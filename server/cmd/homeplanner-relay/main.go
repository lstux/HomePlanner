// homeplanner-relay: relais HomePlanner (voir server/README.md).
package main

import (
	"flag"
	"fmt"
	"log"
	"net/http"
	"os"
	"time"

	"github.com/lstux/homeplanner/server/internal/relay"
)

var version = "dev"

func usage() {
	fmt.Fprintf(os.Stderr, `usage : homeplanner-relay [-config fichier] [serve]
        homeplanner-relay [-config fichier] household add|reset|remove <foyer>
        homeplanner-relay [-config fichier] household list
        homeplanner-relay -version
`)
	os.Exit(2)
}

func main() {
	configPath := flag.String("config", "/etc/homeplanner-relay/relay.json", "fichier de configuration")
	showVersion := flag.Bool("version", false, "affiche la version")
	flag.Usage = usage
	flag.Parse()
	if *showVersion {
		fmt.Println(version)
		return
	}
	cfg, err := relay.LoadConfig(*configPath)
	if err != nil {
		log.Fatal(err)
	}
	args := flag.Args()
	if len(args) == 0 || args[0] == "serve" {
		serve(cfg)
		return
	}
	if args[0] != "household" || len(args) < 2 {
		usage()
	}
	if cfg.Auth.Type != "file" {
		log.Fatal("les foyers se gèrent dans PocketBase avec auth.type=pocketbase ; cette commande ne vaut que pour auth.type=file")
	}
	switch args[1] {
	case "add", "reset":
		if len(args) != 3 {
			usage()
		}
		secret, err := relay.AddHousehold(cfg.Auth.Path, args[2], args[1] == "reset")
		if err != nil {
			log.Fatal(err)
		}
		fmt.Printf("Foyer : %s\nSecret : %s\n(le secret n'est plus affiché ensuite ; à saisir dans la centrale avec l'adresse du relais)\n", args[2], secret)
	case "remove":
		if len(args) != 3 {
			usage()
		}
		if err := relay.RemoveHousehold(cfg.Auth.Path, args[2]); err != nil {
			log.Fatal(err)
		}
	case "list":
		ids, err := relay.ListHouseholds(cfg.Auth.Path)
		if err != nil {
			log.Fatal(err)
		}
		for _, id := range ids {
			fmt.Println(id)
		}
	default:
		usage()
	}
}

func serve(cfg relay.Config) {
	srv := &http.Server{
		Addr:              cfg.Listen,
		Handler:           relay.NewServer(cfg, relay.NewAuthenticator(cfg.Auth)).Handler(),
		ReadHeaderTimeout: 10 * time.Second,
		ReadTimeout:       30 * time.Second,
		WriteTimeout:      time.Duration(cfg.RequestSeconds+cfg.PollSeconds) * time.Second,
		IdleTimeout:       120 * time.Second,
	}
	log.Printf("homeplanner-relay %s à l'écoute sur %s", version, cfg.Listen)
	log.Fatal(srv.ListenAndServe())
}
